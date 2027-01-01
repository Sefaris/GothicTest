#pragma once

namespace gothicTest {

// A revision distinguishes observed pane changes, never an owner. Retain the
// last number on closure so a replacement followed by closure cannot match.
// The comparison key is private and is never dereferenced.
class LootPaneRevision {
    const void* pane_ = nullptr;
    unsigned serial_ = 0;
public:
    // Keep sampling through closed frames until LiveWorld::reset().
    bool tracking() const noexcept { return serial_ != 0; }
    unsigned observe(const void* pane, bool ambiguous) noexcept {
        if (ambiguous || (pane && pane != pane_))
            serial_ = serial_ == 2147483647u ? 1u : serial_ + 1u;
        pane_ = ambiguous ? nullptr : pane;
        return serial_;
    }
};

// Distinguish no external pane from several competing views. Only the
// former can be closure evidence after taking the last stack.
template<class Pane>
struct ExternalPane { Pane* view = nullptr; bool ambiguous = false; };

template<class Link, class Pane>
ExternalPane<Pane> externalPane(Link* first, Pane* hero) {
    ExternalPane<Pane> result;
    for (auto* it = first; it; it = it->next) {
        auto* view = it->data;
        if (!view || view == hero || !view->IsOpen()) continue;
        if (result.view && result.view != view) return {nullptr, true};
        result.view = view;
    }
    return result;
}

template<class Link, class Pane>
Pane* plunderPane(Link* first, Pane* hero, bool plundering) {
    if (!plundering || !hero || !hero->IsOpen()) return nullptr;
    return externalPane(first, hero).view;
}

// currentChest must already have passed the world and reciprocal interaction checks.
template<class Pane, class Chest, class Steal>
bool chestView(Pane* pane, Chest* currentChest, Steal* steal) {
    return pane && currentChest && currentChest->items == pane && pane != steal;
}

// Never dereference a reported owner before finding it in the current world.
// A generic pane cannot be downcast to a steal container by its mode.
template<class Link, class Pane, class Steal, class Npc, class World>
Npc* corpseOwner(Link* first, Pane* pane, Steal* steal, Npc* hero, World* world) {
    if (!pane || !world) return nullptr;
    auto* reported = pane == steal ? steal->GetOwner() : nullptr;
    for (auto* it = first; it; it = it->next) {
        auto* npc = it->data;
        if (!npc || npc == hero) continue;
        if (pane == steal) {
            if (npc != reported) continue;
        } else if (pane != &npc->inventory2 || npc->inventory2.GetOwner() != npc) continue;
        return npc->GetHomeWorld() == world && npc->IsDead() ? npc : nullptr;
    }
    return nullptr;
}

} // namespace gothicTest
