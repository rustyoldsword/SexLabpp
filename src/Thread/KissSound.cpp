#include "KissSound.h"

#include <random>

namespace Thread::KissSound
{
    namespace
    {
        constexpr std::array FILES{
            "Sound\\fx\\SexLab\\fxOral01\\cyupa01.wav",
            "Sound\\fx\\SexLab\\fxOral01\\cyupa02.wav",
            "Sound\\fx\\SexLab\\fxOral01\\cyupa03.wav",
            "Sound\\fx\\SexLab\\fxOral01\\cyupa04.wav",
        };
        constexpr RE::FormID OUTPUT_MODEL{ 0x0D78B4 };  // Skyrim.esm: the one SexLab's own effects use, fades with distance

        // Never the same file twice in a row. Main thread only.
        std::size_t PickFile()
        {
            static std::mt19937 rng{ std::random_device{}() };
            static std::size_t last = 0;
            last = (last + std::uniform_int_distribution<std::size_t>{ 1, FILES.size() - 1 }(rng)) % FILES.size();
            return last;
        }

        bool Start(RE::Actor& a_actor, const char* a_file, float a_volume)
        {
            auto* audio = RE::BSAudioManager::GetSingleton();
            auto* root = a_actor.Get3D();
            if (!audio || !root) {
                return false;
            }
            RE::BSResource::ID id;
            id.GenerateFromPath(a_file);
            RE::BSSoundHandle handle;
            audio->GetSoundHandleByFile(handle, id, 0x1A, 128);
            if (!handle.IsValid()) {
                return false;
            }
            if (const auto* output = RE::TESForm::LookupByID<RE::BGSSoundOutput>(OUTPUT_MODEL)) {
                handle.SetOutputModel(output);
            }
            auto* head = root->GetObjectByName("NPC Head [Head]");
            auto* node = head ? head : root;
            handle.SetPosition(node->world.translate);
            handle.SetObjectToFollow(node);
            handle.SetVolume(a_volume);
            return handle.Play();
        }
    }

    void Play(RE::Actor* a_actor)
    {
        const float volume = std::clamp(Settings::fKissSoundVolume * Settings::fSFXVolume, 0.0f, 1.0f);
        if (!a_actor || volume <= 0.0f) {
            return;
        }
        SKSE::GetTaskInterface()->AddTask([handle = a_actor->GetHandle(), volume]() {
            const auto actor = handle.get();
            if (!actor) {
                return;
            }
            const char* file = FILES[PickFile()];
            const bool played = Start(*actor, file, volume);
            static std::optional<bool> last;
            if (last != played) {
                last = played;
                logger::info("Kiss sound: {} {}, volume {:.2f}", file, played ? "plays" : "did NOT start", volume);
            }
        });
    }
}
