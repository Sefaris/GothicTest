#pragma once
#include <cstdint>
#include <vector>

namespace gothicTest {

// Tightly packed BGRA rows, top to bottom, shared by PNG and MP4 capture.
struct Frame {
    unsigned width, height;
    std::vector<std::uint8_t> pixels;
};

} // namespace gothicTest
