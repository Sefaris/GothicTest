#pragma once
#include "DxCapture.hpp"
#include "Engine.hpp"
#include "Frame.hpp"
#include "VideoRecorder.hpp"

namespace gothicTest::GT_VARIANT {
Frame capture();

// Arm DXGI before Present. Read the same render immediately afterwards,
// even if the runner has disabled PNG screenshots.
template<class Draw>
void renderFrame(bool screenshot, VideoRecorder* video, Draw draw) {
    FrameCapture frame(screenshot || (video && video->hasVideo()));
    if (video) video->beginFrame();
    draw();
    if (video && video->hasVideo()) {
        const auto image = capture();
        video->write(&image);
    } else if (video) video->write(nullptr);
}
}
