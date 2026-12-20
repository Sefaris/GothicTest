#pragma once
#include "Engine.hpp"
#include <string>

namespace gothicTest::GT_VARIANT {

int keyCode(const std::string& name);

class KeyHold {
public:
    explicit KeyHold(int code);
    ~KeyHold();
    static bool pressed(int code);
    static bool active(unsigned short logicalId);
};

} // namespace gothicTest::GT_VARIANT
