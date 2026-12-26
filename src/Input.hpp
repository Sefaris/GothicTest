#pragma once
#include "Engine.hpp"
#include <string>
#include <vector>

namespace gothicTest::GT_VARIANT {

int keyCode(const std::string& name);
int menuWheelCode(const std::string& name);

class KeyHold {
    std::vector<int> codes_;
public:
    explicit KeyHold(int code);
    explicit KeyHold(std::vector<int> codes);
    ~KeyHold();
    KeyHold(const KeyHold&) = delete;
    KeyHold& operator=(const KeyHold&) = delete;
    void dispatch() const;
    static bool pressed(int code);
    static bool keyEdge(int code);
    static bool actionEdge(unsigned short logicalId);
    static void endFrame();
    static bool active(unsigned short logicalId);
};

class MouseMove {
public:
    MouseMove(int dx, int dy, int wheel = 0);
    ~MouseMove();
    MouseMove(const MouseMove&) = delete;
    MouseMove& operator=(const MouseMove&) = delete;
    static bool read(float& x, float& y, float& wheel);
};

} // namespace gothicTest::GT_VARIANT
