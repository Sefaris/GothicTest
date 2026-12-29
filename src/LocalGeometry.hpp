#pragma once
#include <cmath>
#include <string_view>

namespace gothicTest::localGeometry {
constexpr int range = 350;
constexpr int arcSteps = 6;
constexpr float arcReach = 135.f;

// Anchors are measured separately from the forward discovery radius. A visible
// point might be farther away, on another storey or across an impassable drop.
inline bool withinReach(float horizontal, float vertical) noexcept {
    return horizontal >= 0.f && std::abs(vertical) <= 160.f &&
        std::hypot(horizontal, vertical) <= range;
}

inline const char* surface(const char* kind, bool object) noexcept {
    if (!kind) return nullptr;
    const std::string_view value(kind);
    // Closed allowlist. Identity, occupancy and access are never ring data.
    return !object && (value == "step" || value == "cliff" || value == "slope")
        ? kind : "solid";
}

template<class Clear>
bool arcClear(float heading, int milliRadians, Clear clear) {
    if (!std::isfinite(heading) || milliRadians < -500 || milliRadians > 500) return false;
    const float delta = float(milliRadians) * .001f;
    const float margin = std::copysign(.1f, delta);
    for (int i = 0; i <= arcSteps; ++i) {
        const float candidate = heading + (delta + margin) * (float(i) / float(arcSteps));
        if (!clear(candidate)) return false;
    }
    return true;
}
}
