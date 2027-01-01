#include "PropTracker.h"

#include "PropSlots.h"
#include "SkinBone.h"

namespace Thread::Interaction::NiSurface::Geometry
{
    namespace
    {
        // Props are a few thousand vertices; anything bigger is furniture or a creature part and not worth measuring.
        constexpr std::uint32_t MAX_VERTICES{ 20000 };

        NiSurface::Prop::Vec ToVec(const RE::NiPoint3& a_point) { return { a_point.x, a_point.y, a_point.z }; }
        RE::NiPoint3 ToPoint(const NiSurface::Prop::Vec& a_vec) { return { a_vec.x, a_vec.y, a_vec.z }; }

        // Vertex positions in the mesh's own space. Empty when the mesh has no readable vertex buffer.
        std::vector<RE::NiPoint3> ReadPositions(const RE::BSGraphics::VertexDesc& a_desc, const std::uint8_t* a_data, std::uint32_t a_count)
        {
            std::vector<RE::NiPoint3> result;
            auto desc = a_desc;
            const auto stride = desc.GetSize();
            if (!a_data || a_count == 0 || a_count > MAX_VERTICES || !desc.HasFlag(RE::BSGraphics::Vertex::Flags::VF_VERTEX) || stride < sizeof(float) * 3) {
                return result;
            }
            result.reserve(a_count);
            for (std::uint32_t i = 0; i < a_count; ++i) {
                const auto* position = reinterpret_cast<const float*>(a_data + static_cast<std::size_t>(i) * stride);
                result.emplace_back(position[0], position[1], position[2]);
            }
            return result;
        }

        // Skinned props keep their bones inside their own nif: take the current pose, relative to the AnimObject node.
        std::vector<RE::NiPoint3> ReadSkinned(RE::BSGeometry* a_geometry, const RE::NiAVObject* a_node)
        {
            auto* skin = a_geometry->GetGeometryRuntimeData().skinInstance.get();
            auto* skinData = skin ? skin->skinData.get() : nullptr;
            auto* partition = skin ? skin->skinPartition.get() : nullptr;
            if (!skinData || !partition || partition->numPartitions == 0 || !partition->partitions[0].buffData) {
                return {};
            }
            const auto local = ReadPositions(partition->partitions[0].vertexDesc, partition->partitions[0].buffData->rawVertexData, partition->vertexCount);
            if (local.empty()) {
                return {};
            }
            std::vector<RE::NiPoint3> world(local.size());
            std::vector<float> weights(local.size(), 0.0f);
            const auto boneCount = std::min(skin->numMatrices, skinData->GetBoneCount());
            for (std::uint32_t i = 0; i < boneCount; ++i) {
                const auto* vertices = skinData->GetBoneDataBoneVertData(i);
                const auto bone = Detail::ResolveSkinBone(skin, static_cast<std::uint16_t>(i));
                const auto* boneWorld = bone.GetWorld();
                if (!vertices || !boneWorld) {
                    continue;
                }
                const auto transform = *boneWorld * skinData->GetBoneDataSkinToBone(i);
                for (std::uint16_t k = 0; k < skinData->GetBoneDataVerts(i); ++k) {
                    const auto& vertex = vertices[k];
                    if (vertex.vert < local.size()) {
                        world[vertex.vert] += (transform * local[vertex.vert]) * vertex.weight;
                        weights[vertex.vert] += vertex.weight;
                    }
                }
            }
            const auto toNode = a_node->world.Invert();
            std::vector<RE::NiPoint3> result;
            result.reserve(local.size());
            for (std::size_t i = 0; i < local.size(); ++i) {
                if (weights[i] > 0.5f) {
                    result.push_back(toNode * (world[i] / weights[i]));
                }
            }
            return result;
        }

        ShaftShape MakeShape(const RE::NiTransform& a_world, const NiSurface::Prop::Profile& a_profile, bool a_reversed)
        {
            ShaftShape shape;
            shape.sections.reserve(a_profile.sections.size());
            for (const auto& section : a_profile.sections) {
                shape.sections.push_back({ a_world * ToPoint(section.center), section.radius * a_world.scale });
            }
            if (a_reversed) {
                std::ranges::reverse(shape.sections);
            }
            shape.tip = a_world * ToPoint(a_reversed ? a_profile.front : a_profile.back);
            shape.size = { a_profile.length * a_world.scale, a_profile.radius * a_world.scale };
            return shape;
        }
    }

    void PropTracker::Track(RE::Actor* a_owner, Slot& a_slot, RE::NiAVObject* a_object, std::uint8_t a_source, bool a_logRejected)
    {
        std::vector<RE::NiPointer<RE::BSGeometry>> current;
        if (a_object && !a_object->GetFlags().any(RE::NiAVObject::Flag::kHidden)) {
            RE::BSVisit::TraverseScenegraphGeometries(a_object, [&](RE::BSGeometry* a_geometry) {
                current.emplace_back(a_geometry);
                return RE::BSVisit::BSVisitControl::kContinue;
            });
        }
        if (current != a_slot.geometries) {
            a_slot.geometries = std::move(current);
            a_slot.tracked.clear();
            a_slot.measured = false;
            return;  // measured on the next frame: the bones inside a new prop have no world position yet
        }
        if (!a_slot.measured) {
            a_slot.measured = true;
            for (const auto& geometry : a_slot.geometries) {
                const auto& runtime = geometry->GetGeometryRuntimeData();
                if (!runtime.shaderProperty || netimmerse_cast<RE::BSEffectShaderProperty*>(runtime.shaderProperty.get())) {
                    continue;  // cum, glow and smoke are not solid
                }
                if (NiSurface::Prop::IsExcludedName(std::string_view(geometry->name.c_str()))) {
                    continue;
                }
                Tracked entry;
                std::vector<RE::NiPoint3> points;
                if (runtime.skinInstance) {
                    entry.frame.reset(a_object);
                    points = ReadSkinned(geometry.get(), a_object);
                } else if (auto* shape = geometry->AsTriShape(); shape && runtime.rendererData) {
                    entry.frame.reset(geometry.get());
                    points = ReadPositions(runtime.vertexDesc, runtime.rendererData->rawVertexData, shape->GetTrishapeRuntimeData().vertexCount);
                }
                if (points.empty()) {
                    continue;
                }
                std::vector<NiSurface::Prop::Vec> vertices;
                vertices.reserve(points.size());
                std::ranges::transform(points, std::back_inserter(vertices), ToVec);
                auto profile = NiSurface::Prop::BuildProfile(vertices, entry.frame->world.scale);
                if (profile || a_logRejected) {
                    logger::info("NiSurface Interaction: Prop '{}' on {} of actor {:X}: {}", geometry->name,
                        a_logRejected || !a_object->parent ? a_object->name : a_object->parent->name, a_owner->GetFormID(),
                        profile ? std::format("length={:.1f}, radius={:.2f}", profile->length * entry.frame->world.scale, profile->radius * entry.frame->world.scale) :
                                  std::string{ "not a penetrating shape" });
                }
                if (profile) {
                    entry.profile = std::move(*profile);
                    a_slot.tracked.push_back(std::move(entry));
                }
            }
        }
        for (const auto& entry : a_slot.tracked) {
            const auto& world = entry.frame->world;
            props.push_back({ a_source, MakeShape(world, entry.profile, false), MakeShape(world, entry.profile, true),
                entry.profile.backClosed, entry.profile.frontClosed });
        }
    }

    static_assert(sizeof(decltype(RE::AnimationObjects::animationObjects)::value_type) == 0x28, "records are stored inline, not as pointers");

    void PropTracker::Update(RE::Actor* a_owner, const std::array<RE::NiNode*, NODE_COUNT>& a_nodes)
    {
        props.clear();
        for (std::size_t i = 0; i < NODE_COUNT; ++i) {
            Track(a_owner, slots[i], a_nodes[i], static_cast<std::uint8_t>(10 + i), true);
        }

        // The game keeps every prop it has attached in one list. Whose it is follows from the scene graph.
        std::vector<RE::NiPointer<RE::NiAVObject>> found;
        const RE::NiAVObject* root = a_owner->Get3D();
        if (auto* manager = RE::AnimationObjects::GetSingleton(); manager && root) {
            RE::BSSpinLockGuard guard(manager->lock);
            for (const auto& entry : manager->animationObjects) {
                if (entry.attachedObject && NiSurface::Prop::HangsElsewhere<RE::NiAVObject>(entry.attachedObject.get(), root, a_nodes)) {
                    found.push_back(entry.attachedObject);
                }
            }
        }
        NiSurface::Prop::KeepSlots(elsewhere, found);
        for (std::size_t i = 0; i < ELSEWHERE_COUNT; ++i) {
            // Furniture comes in dozens of parts: only those that can penetrate are worth a line in the log
            Track(a_owner, slots[NODE_COUNT + i], elsewhere[i].get(), static_cast<std::uint8_t>(10 + NODE_COUNT + i), false);
        }
    }
}
