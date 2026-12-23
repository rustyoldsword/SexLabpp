#include "OAAArms.h"

#include "ArmSteady.h"

#include <array>
#include <unordered_map>

namespace Integration::OAAArms
{
    namespace
    {
        // Moved by every body animation and by no arm or alignment mod: they tell whether the animation ran
        constexpr std::array<const char*, 2> witnessNames{ "NPC COM [COM ]", "NPC Pelvis [Pelv]" };
        constexpr std::array<std::array<const char*, 4>, 2> armNames{ {
            { "NPC L Clavicle [LClv]", "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]", "NPC L Hand [LHnd]" },
            { "NPC R Clavicle [RClv]", "NPC R UpperArm [RUar]", "NPC R Forearm [RLar]", "NPC R Hand [RHnd]" },
        } };

        struct Witness
        {
            RE::NiPointer<RE::NiAVObject> node;
            RE::NiTransform last;
        };

        struct State
        {
            RE::NiPointer<RE::NiAVObject> root;
            std::array<Witness, 2> witnesses;
            std::array<ArmSteady::Arm, 2> arms;
            bool present{ false };
        };

        std::unordered_map<RE::FormID, State> states{};  // main thread only

        void CollectBones(RE::NiAVObject* a_node, const std::array<RE::NiAVObject*, 4>& a_named, std::vector<RE::NiAVObject*>& a_out)
        {
            const auto node = a_node->AsNode();
            if (!node) {
                return;
            }
            for (const auto& child : node->GetChildren()) {
                if (!child) {
                    continue;
                }
                if (std::ranges::find(a_named, child.get()) == a_named.end() && ArmSteady::IsSkeletonBone(child->name.c_str())) {
                    a_out.push_back(child.get());
                }
                CollectBones(child.get(), a_named, a_out);
            }
        }

        void Bind(State& a_state, RE::Actor* a_actor, RE::NiAVObject* a_root)
        {
            a_state = {};
            a_state.root.reset(a_root);
            for (std::size_t i = 0; i < witnessNames.size(); ++i) {
                a_state.witnesses[i].node.reset(a_root->GetObjectByName(witnessNames[i]));
            }
            int bound = 0;
            for (std::size_t side = 0; side < armNames.size(); ++side) {
                std::array<RE::NiAVObject*, 4> named{};
                std::ranges::transform(armNames[side], named.begin(), [&](const char* a_name) { return a_root->GetObjectByName(a_name); });
                std::vector<RE::NiAVObject*> below;
                if (named[0]) {
                    CollectBones(named[0], named, below);
                }
                bound += a_state.arms[side].Bind(named, below);
            }
            logger::info("Arms {:X}: kept steady around OStim Anchor Align ({} arm(s), {} bones)", a_actor->GetFormID(), bound,
                a_state.arms[0].bones.size() + a_state.arms[1].bones.size());
        }

        bool BodyStill(const State& a_state)
        {
            return std::ranges::all_of(a_state.witnesses, [](const Witness& w) { return w.node && w.node->local == w.last; });
        }

        void LetGo(RE::FormID a_id, State& a_state)
        {
            for (auto& arm : a_state.arms) {
                arm.Release();
            }
            const auto& [left, right] = a_state.arms;
            logger::info("Arms {:X}: scene over. Frames {}; animation had not written the arm in L {} / R {} (its pose was put back), mark in doubt {} / {}; "
                         "corrected arm eased in {} / {} frames, largest elbow hop asked for {:.0f} / {:.0f} deg",
                a_id, std::max(left.frames, right.frames), left.restored, right.restored, left.doubtful, right.doubtful, left.eased, right.eased,
                left.worstHop * 57.29578f, right.worstHop * 57.29578f);
        }
    }

    void Before(const std::vector<RE::NiPointer<RE::Actor>>& a_actors)
    {
        if (a_actors.empty() && states.empty()) {
            return;
        }
        for (auto& [id, state] : states) {
            state.present = false;
        }
        for (const auto& pointer : a_actors) {
            const auto actor = pointer.get();
            const auto root = actor ? actor->Get3D(false) : nullptr;
            if (!root) {
                continue;
            }
            auto& state = states[actor->GetFormID()];
            if (state.root.get() != root) {  // first frame, or the 3D was loaded again
                Bind(state, actor, root);
            }
            state.present = true;
            const bool still = BodyStill(state);
            for (auto& arm : state.arms) {
                arm.Before(still);
            }
        }
        std::erase_if(states, [](auto& a_entry) {
            if (a_entry.second.present) {
                return false;
            }
            LetGo(a_entry.first, a_entry.second);
            return true;
        });
    }

    void After(float a_delta)
    {
        for (auto& [id, state] : states) {
            for (auto& arm : state.arms) {
                arm.After(a_delta);
            }
            for (auto& witness : state.witnesses) {
                if (witness.node) {
                    witness.last = witness.node->local;
                }
            }
        }
    }
}
