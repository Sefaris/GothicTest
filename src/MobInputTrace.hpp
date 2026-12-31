#pragma once
#include <cstddef>
#include <cstdint>

namespace gothicTest {
// Verified stock G2A 2.6 call to virtual GetState(GAME_DOWN) in
// CheckMobInteraction, before its result is forwarded to ordinary Interact.
inline constexpr std::uintptr_t ravenMobDownReturn = 0x00698624u;
inline constexpr unsigned char ravenMobDownBytes[] = {0x6a,0x04,0x89,0x44,0x24,0x1c,0xff,0x52,0x04};
constexpr bool matchesRavenMobDownBytes(const unsigned char* bytes, std::size_t count) noexcept {
    if (!bytes || count != sizeof ravenMobDownBytes) return false;
    for (std::size_t i = 0; i < count; ++i)
        if (bytes[i] != ravenMobDownBytes[i]) return false;
    return true;
}
constexpr bool mobReadAtVerifiedSite(std::uintptr_t caller, bool active, bool own, bool supported) noexcept {
    return caller == ravenMobDownReturn && active && own && supported;
}
struct MobInputTrace {
    bool readThisFrame = false;
    std::uint64_t reads = 0;
    std::uint64_t frames = 0;
    double seconds = 0.0;
    void beginFrame() noexcept { readThisFrame = false; }
    void read(bool verified) noexcept {
        if (!verified) return;
        ++reads;
        readThisFrame = true;
    }
    void finishFrame(float elapsed) noexcept {
        if (readThisFrame && elapsed > 0) {
            ++frames;
            seconds += elapsed;
        }
        readThisFrame = false;
    }
};
}