#include "OpeningDriver.h"

#include "Integration/CbpcApi.h"

namespace Thread::Interaction::NiSurface
{
    namespace
    {
        // CBPC writes these bones every frame. The four vulva bones are entries of their own; the four anus bones all belong to
        // one entry named "Anal" (Thing::updateAnal), and stopping them by bone name does nothing.
        void SetCbpc(RE::Actor* a_actor, bool a_vagina, bool a_run)
        {
            auto* cbpc = Integration::Cbpc::Acquire();
            if (!cbpc || !a_actor) {
                return;
            }
            const auto set = [&](const char* a_entry) {
                a_run ? cbpc->StartPhysics(a_actor, a_entry) : cbpc->StopPhysics(a_actor, a_entry);
            };
            if (!a_vagina) {
                set("Anal");
                return;
            }
            for (const auto& direction : OpeningMath::VAGINA) {
                set(direction.node);
            }
        }

        void Move(RE::NiNode* a_node, const std::array<float, 3>& a_position)
        {
            a_node->local.translate = { a_position[0], a_position[1], a_position[2] };
            RE::NiUpdateData update{ 0.0f, RE::NiUpdateData::Flag::kNone };
            a_node->Update(update);
        }
    }

    OpeningDriver::OpeningDriver(RE::Actor* a_actor) :
      actor(a_actor->GetHandle())
    {
        auto* root = a_actor->Get3D();
        const auto* race = a_actor->GetRace();
        const auto* raceId = race ? race->GetFormEditorID() : nullptr;
        const bool ube = raceId && std::string_view(raceId).contains("UBE");
        for (const bool vagina : { true, false }) {
            auto& orifice = orifices[vagina ? 0 : 1];
            orifice.vagina = vagina;
            orifice.gape = OpeningMath::GetGape(vagina, ube);
            for (const auto& direction : vagina ? OpeningMath::VAGINA : OpeningMath::ANUS) {
                auto* object = root ? root->GetObjectByName(direction.node) : nullptr;
                if (auto* node = object ? object->AsNode() : nullptr) {
                    orifice.bones.push_back({ RE::NiPointer{ node }, std::addressof(direction), {} });
                }
            }
        }
    }

    void OpeningDriver::Update(const Hole& a_vagina, const Hole& a_anus, float a_delta)
    {
        Drive(orifices[0], a_vagina, a_delta);
        Drive(orifices[1], a_anus, a_delta);
    }

    void OpeningDriver::Drive(Orifice& a_orifice, const Hole& a_hole, float a_delta)
    {
        const auto a_radius = a_hole.propRadius;
        if (a_orifice.bones.empty() || (!a_orifice.active && a_radius <= 0.0f)) {
            return;
        }
        const auto owner = actor.get();
        if (!a_orifice.active) {
            a_orifice.active = true;
            a_orifice.report = {};
            a_orifice.grip = {};
            SetCbpc(owner.get(), a_orifice.vagina, false);
            logger::info("NiSurface Interaction: Opening {} of actor {:X} around a prop, radius={:.2f}, bone travel up to {:.1f}, scale={:.2f}, CBPC={}",
                a_orifice.vagina ? "vagina" : "anus", owner ? owner->GetFormID() : 0, a_radius, a_orifice.gape.limit, Settings::fPropOpeningScale,
                Integration::Cbpc::Acquire() != nullptr);
        }
        const auto target = OpeningMath::TargetTravel(a_radius, a_orifice.gape, Settings::fPropOpeningScale);
        a_orifice.travel = OpeningMath::Approach(a_orifice.travel, target, a_delta);
        // Closed again: the bones go back exactly to rest, whatever is left of the grip
        const auto grip = a_orifice.travel > 0.0f ? a_orifice.grip.Follow(a_radius > 0.0f, a_hole.propDepth, a_delta) * std::clamp(Settings::fPropGripScale, 0.0f, 3.0f) : 0.0f;
        const auto overwritten = std::ranges::any_of(a_orifice.bones, [](const Bone& a_bone) {
            const auto& local = a_bone.node->local.translate;
            return a_bone.tracker.Overwritten({ local.x, local.y, local.z });
        });
        auto& report = a_orifice.report;
        report.gripIn = std::max(report.gripIn, grip);
        report.gripOut = std::min(report.gripOut, grip);
        const auto due = report.Add(overwritten, a_orifice.travel, a_hole.skinRadius, a_delta);
        if (due || a_orifice.travel <= 0.0f) {
            logger::info("NiSurface Interaction: {} of actor {:X} {}: skin radius {:.2f} -> {:.2f}, bone travel {:.1f}, rim dragged {:.2f} in / {:.2f} out, {} frames, bones moved by another mod in {}",
                a_orifice.vagina ? "Vagina" : "Anus", owner ? owner->GetFormID() : 0, due ? "open for a second" : "closed", report.skinClosed, report.skinWidest,
                report.travelWidest, report.gripIn, -report.gripOut, report.frames, report.overwritten);
        }
        for (auto& bone : a_orifice.bones) {
            const auto& local = bone.node->local.translate;
            const auto travel = a_orifice.travel;
            RE::NiPoint3 drag{};  // skin along the canal -> bone travel in the parent's space
            if (const auto* parent = bone.node->parent; parent && grip != 0.0f) {
                drag = parent->world.rotate.Transpose() * a_hole.axis * (grip * a_orifice.gape.perRadius);
            }
            Move(bone.node.get(), bone.tracker.Apply({ local.x, local.y, local.z },
                                      { bone.direction->x * travel + drag.x, bone.direction->y * travel + drag.y, bone.direction->z * travel + drag.z }));
        }
        if (a_orifice.travel <= 0.0f) {
            a_orifice.active = false;
            for (auto& bone : a_orifice.bones) {
                bone.tracker = {};
            }
            SetCbpc(owner.get(), a_orifice.vagina, true);
        }
    }

    // The scene can be destroyed from a Papyrus thread, so the bones are put back by a task on the main thread.
    void OpeningDriver::Release()
    {
        std::vector<std::pair<RE::NiPointer<RE::NiNode>, OpeningMath::Tracker>> bones;
        bool vagina = false, anus = false;
        for (auto& orifice : orifices) {
            if (!orifice.active) {
                continue;
            }
            orifice.active = false;
            (orifice.vagina ? vagina : anus) = true;
            for (auto& bone : orifice.bones) {
                bones.emplace_back(bone.node, bone.tracker);
            }
        }
        if (bones.empty()) {
            return;
        }
        SKSE::GetTaskInterface()->AddTask([handle = actor, bones = std::move(bones), vagina, anus]() {
            for (const auto& [node, tracker] : bones) {
                const auto& local = node->local.translate;
                if (tracker.valid && std::array{ local.x, local.y, local.z } == tracker.written) {
                    Move(node.get(), tracker.rest);
                }
            }
            const auto owner = handle.get();
            if (vagina) {
                SetCbpc(owner.get(), true, true);
            }
            if (anus) {
                SetCbpc(owner.get(), false, true);
            }
        });
    }
}
