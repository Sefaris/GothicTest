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
    FrameCapture frame(screenshot || video);
    if (video) video->beginFrame();
    draw();
    if (video) video->write(capture());
}
}
