#pragma once

namespace gothicTest {

// G1 has no per-pane invMode. Never infer plunder merely from a second
// inventory, and never choose between multiple external views.
template<class Link, class Pane>
Pane* plunderPane(Link* first, Pane* hero, bool plundering) {
    if (!plundering || !hero || !hero->IsOpen()) return nullptr;
    Pane* result = nullptr;
    for (auto* it = first; it; it = it->next) {
        auto* view = it->data;
        if (!view || view == hero || !view->IsOpen()) continue;
        if (result && result != view) return nullptr;
        result = view;
    }
    return result;
}

} // namespace gothicTest
