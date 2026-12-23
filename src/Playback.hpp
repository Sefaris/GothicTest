#pragma once
#include <chrono>

namespace gothicTest {

// Keep the physics step independent of the wall-clock playback multiplier.
constexpr int defaultTimeMultiplier = 5;
constexpr int timeMultiplier(char option) {
    return option >= '1' && option <= '8' ? option - '0' : defaultTimeMultiplier;
}

constexpr auto frameInterval(int multiplier, int fps = 40) {
    return std::chrono::microseconds(1000000 / fps / multiplier);
}

// Gothic applies frame time to mouse deltas a second time. Match 60 Hz
// rotation above 60 FPS. Bound the gain for very short or missing samples.
constexpr float mouseGain(float frameMs) {
    constexpr float referenceMs = 1000.f / 60.f;
    if (!(frameMs > 0 && frameMs < referenceMs)) return 1.f;
    return referenceMs / (frameMs < 1.f ? 1.f : frameMs);
}

} // namespace gothicTest
