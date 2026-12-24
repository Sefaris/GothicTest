#pragma once
#include "Engine.hpp"
#include <string>
#include <vector>

namespace gothicTest::GT_VARIANT {

int keyCode(const std::string& name);

class KeyHold {
    bool firstFrame_ = true;
    std::vector<int> codes_;
    std::vector<unsigned short> actions_;
public:
    explicit KeyHold(int code);
    explicit KeyHold(std::vector<int> codes);
    ~KeyHold();
    KeyHold(const KeyHold&) = delete;
    KeyHold& operator=(const KeyHold&) = delete;
    void dispatch() const;
    static bool pressed(int code);
    static bool combined(unsigned short logicalId);
    static bool firstFrame();
    static void endFrame();
    static bool active(unsigned short logicalId);
};

} // namespace gothicTest::GT_VARIANT
