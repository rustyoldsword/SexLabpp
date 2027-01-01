#pragma once

// CBPC's plugin interface, revision 1 (CBPC 1.8.0 and later).
// Method order and signatures must match CBPC's own vtable exactly: see work\AutoBreastColliders\RE.md, section 1.
namespace Integration::Cbpc
{
    inline constexpr std::uint32_t kConfigIndex = 0xFFFFFFFF;  // index carried by colliders that came from config files
    inline constexpr std::uint32_t kSphere = 0;
    inline constexpr std::uint32_t kCapsule = 1;

    struct Interface001
    {
        virtual std::uint32_t getBuildNumber() = 0;
        virtual const char*   GetVersion() = 0;
        virtual const char*   GetVersionMinor() = 0;
        virtual const char*   GetVersionBeta() = 0;
        virtual void          ReloadConfig() = 0;
        virtual void          StartPhysics(RE::Actor* a_actor, const char* a_node) = 0;
        virtual void          StopPhysics(RE::Actor* a_actor, const char* a_node) = 0;
        virtual bool          AttachColliderSphere(RE::Actor* a_actor, const char* a_node, RE::NiPoint3 a_position, float a_radius, float a_scaleWeight, std::uint32_t a_index, bool a_affectedNode) = 0;
        virtual bool          AttachColliderCapsule(RE::Actor* a_actor, const char* a_node, RE::NiPoint3 a_end1, float a_radius1, RE::NiPoint3 a_end2, float a_radius2, float a_scaleWeight, std::uint32_t a_index, bool a_affectedNode) = 0;
        virtual bool          DetachCollider(RE::Actor* a_actor, const char* a_node, std::uint32_t a_type, std::uint32_t a_index, bool a_affectedNode) = 0;
        virtual void          ApplyCollisionInterpolation(RE::Actor* a_actor, const char* a_uniqueName, std::uint32_t a_percentage) = 0;
        virtual void          ApplyBounceInterpolation(RE::Actor* a_actor, const char* a_uniqueName, std::uint32_t a_percentage) = 0;
        virtual void          RefreshActorBounceSettings(RE::Actor* a_actor) = 0;
        virtual void          RefreshActorCollisionSettings(RE::Actor* a_actor) = 0;
        virtual void          ReloadSystemConfig() = 0;
        virtual void          PausePhysics() = 0;
        virtual void          ResumePhysics() = 0;
    };

    // Call at kPostPostLoad or later. Returns nullptr when CBPC is missing or older than 1.8.0.
    Interface001* Acquire();
}
