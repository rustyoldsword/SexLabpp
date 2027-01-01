#pragma once

// Dwemer: bookkeeping for props an animation hangs on bones other than the four AnimObject nodes (hand, pelvis, furniture root).
// Plain logic without CommonLib, tested offline by tests/PropSlotsTest.cpp.

#include <algorithm>
#include <array>
#include <vector>

namespace Thread::Interaction::NiSurface::Prop
{
    // True when the object belongs to the scene graph under a_root and does not hang on one of the watched nodes.
    template <class Node, class Watched>
    bool HangsElsewhere(const Node* a_object, const Node* a_root, const Watched& a_watched)
    {
        if (!a_object || !a_root || a_object == a_root) {
            return false;
        }
        for (const Node* node = a_object; node; node = node->parent) {
            if (node == a_root) {
                return true;
            }
            if (std::ranges::any_of(a_watched, [&](const auto* a_node) { return static_cast<const Node*>(a_node) == node; })) {
                return false;
            }
        }
        return false;
    }

    // Puts the found props into numbered slots. A prop keeps its number for as long as it is found; what does not fit is dropped.
    template <class T, std::size_t N, class Range>
    void KeepSlots(std::array<T, N>& a_slots, const Range& a_found)
    {
        for (auto& slot : a_slots) {
            if (std::ranges::find(a_found, slot) == std::ranges::end(a_found)) {
                slot = T{};
            }
        }
        for (const auto& object : a_found) {
            if (std::ranges::find(a_slots, object) == a_slots.end()) {
                if (const auto free = std::ranges::find(a_slots, T{}); free != a_slots.end()) {
                    *free = object;
                }
            }
        }
    }
}
