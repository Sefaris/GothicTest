#pragma once
#include "Frame.hpp"

namespace gothicTest {

void initDxCapture();
bool hasDxFrame();
Frame captureDxFrame();

struct FrameCapture {
    explicit FrameCapture(bool record);
    ~FrameCapture();
};

} // namespace gothicTest
