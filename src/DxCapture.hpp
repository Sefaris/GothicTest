#pragma once
#include "Protocol.hpp"

namespace gothicTest {

void initDxCapture();
bool hasDxFrame();
Reply captureDxFrame();

struct FrameCapture {
    explicit FrameCapture(bool record);
    ~FrameCapture();
};

} // namespace gothicTest
