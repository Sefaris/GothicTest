#pragma once

namespace gothicTest {
// Both supported SDKs use these values and mask. Pointer presence wins even
// if the animation controller has not updated its body state yet.
constexpr bool mobBodyBlocked(int bodyState) noexcept {
    const int base = bodyState & 31;
    return base == 11 || base == 12 || base == 15 || base == 16;
}
constexpr bool mobSaveBlocked(bool hasMob, int bodyState) noexcept {
    return hasMob || mobBodyBlocked(bodyState);
}
}
