#pragma once
#include <cstdint>
#include <vector>

namespace gothicTest {

// Tightly packed BGRA rows, top to bottom, shared by PNG and MP4 capture.
enum class FrameSource { Unknown, NativeFront, DxgiBack };

struct Frame {
    unsigned width, height;
    std::vector<std::uint8_t> pixels;
    FrameSource source = FrameSource::Unknown;
};

} // namespace gothicTest
