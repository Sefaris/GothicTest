#pragma once

namespace gothicTest {
// Never call into a candidate from the NPC until it matches a current world
// member. A reservation, another occupant or a stale pointer is not proof.
template<class Node, class Pointer, class Confirm>
auto confirmedMob(Node* first, Pointer current, Confirm confirm) -> Pointer {
    if (current) for (auto* it = first; it; it = it->next) {
        if (it->data == current) return confirm(it->data);
    }
    return nullptr;
}
}
